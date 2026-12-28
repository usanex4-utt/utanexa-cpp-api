
pipeline {
    agent any

    options {
        timestamps()
        disableConcurrentBuilds()
    }

    environment {
        IMAGE_NAME = 'utanexa-cpp-api'
        IMAGE_TAG = "${BUILD_NUMBER}"
    }

    stages {

        stage('Checkout') {
            steps {
                checkout scm
            }
        }

        stage('Check Tools') {
            steps {
                bat '''
                    git --version
                    docker --version
                    docker info
                '''
            }
        }

        stage('Docker Build') {
            steps {
                bat '''
                    docker build -t %IMAGE_NAME%:%IMAGE_TAG% .
                    if errorlevel 1 exit /b 1
                '''
            }
        }

        stage('Verify Image') {
            steps {
                bat '''
                    docker image inspect %IMAGE_NAME%:%IMAGE_TAG%
                '''
            }
        }
    }

    post {
        success {
            echo 'UtaNexa C++ API build successful!'
        }

        failure {
            echo 'Build failed. Check Console Output.'
        }

        always {
            archiveArtifacts artifacts: 'build/utanexa_cpp_api',
                             allowEmptyArchive: true
        }
    }
}
